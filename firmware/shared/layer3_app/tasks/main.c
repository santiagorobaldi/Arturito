



void taskTestEncoder(params)
{
    q_supervisora = *params;
}

void init()
{
    sistema_base_init();

    q_entrada();

    taskCreate(taskTestEncoder,QueuHandler_t q_entrada);
}